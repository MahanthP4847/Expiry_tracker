#include "engine_api.h"
#include "common.h"
#include "date_utils.h"
#include "item.h"
#include "inventory.h"
#include "analytics.h"
#include "storage.h"
#include "ds_linear.h"
#include "ds_trees.h"
#include "ds_graph_hash.h"
#include <stdarg.h>
#ifdef _WIN32
#include <direct.h>
#endif

static Inventory g_inv;
static bool g_initialized = false;

/* =========================================================================
 * DYNAMIC JSON STRING BUILDER & SIMPLE FLAT JSON PARSER
 * ========================================================================= */

typedef struct {
    char *buf;
    size_t len;
    size_t cap;
} JsonBuf;

static void jb_init(JsonBuf *jb) {
    jb->cap = 4096;
    jb->len = 0;
    jb->buf = (char *)malloc(jb->cap);
    if (jb->buf) jb->buf[0] = '\0';
}

static void jb_ensure(JsonBuf *jb, size_t extra) {
    if (!jb->buf) return;
    if (jb->len + extra + 1 <= jb->cap) return;
    size_t new_cap = jb->cap * 2;
    while (new_cap < jb->len + extra + 1) new_cap *= 2;
    char *tmp = (char *)realloc(jb->buf, new_cap);
    if (tmp) {
        jb->buf = tmp;
        jb->cap = new_cap;
    }
}

static void jb_append(JsonBuf *jb, const char *s) {
    if (!s || !jb->buf) return;
    size_t slen = strlen(s);
    jb_ensure(jb, slen);
    if (jb->len + slen < jb->cap) {
        memcpy(jb->buf + jb->len, s, slen + 1);
        jb->len += slen;
    }
}

static void jb_appendf(JsonBuf *jb, const char *fmt, ...) {
    if (!jb->buf) return;
    va_list args, args_cp;
    va_start(args, fmt);
    va_copy(args_cp, args);
    int needed = vsnprintf(NULL, 0, fmt, args);
    va_end(args);
    if (needed > 0) {
        jb_ensure(jb, (size_t)needed);
        if (jb->len + (size_t)needed < jb->cap) {
            vsnprintf(jb->buf + jb->len, jb->cap - jb->len, fmt, args_cp);
            jb->len += (size_t)needed;
        }
    }
    va_end(args_cp);
}

static void jb_append_json_str(JsonBuf *jb, const char *s) {
    jb_append(jb, "\"");
    if (s) {
        for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
            unsigned char c = *p;
            if (c == '\"') jb_append(jb, "\\\"");
            else if (c == '\\') jb_append(jb, "\\\\");
            else if (c == '\n') jb_append(jb, "\\n");
            else if (c == '\r') jb_append(jb, "\\r");
            else if (c == '\t') jb_append(jb, "\\t");
            else if (c < 0x20) jb_appendf(jb, "\\u%04x", c);
            else {
                char ch[2] = {(char)c, '\0'};
                jb_append(jb, ch);
            }
        }
    }
    jb_append(jb, "\"");
}

static char *jb_status_json(bool ok, const char *msg) {
    JsonBuf jb;
    jb_init(&jb);
    jb_append(&jb, "{\"ok\":");
    jb_append(&jb, ok ? "true" : "false");
    jb_append(&jb, ",\"message\":");
    jb_append_json_str(&jb, msg ? msg : "");
    jb_append(&jb, "}");
    return jb.buf;
}

static void jb_autosave(void) {
    save_inventory(&g_inv, "inventory.csv");
    save_budgets(&g_inv, "budgets.csv");
    save_logs(&g_inv, "audit.log");
    save_graph_edges(&g_inv, "graph_edges.csv");
}

static bool json_get_str(const char *json, const char *key, char *out, size_t out_sz) {
    if (!json || !key || !out || out_sz == 0) return false;
    out[0] = '\0';
    char pat[128];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *p = strstr(json, pat);
    if (!p) return false;
    p += strlen(pat);
    while (*p && (*p == ' ' || *p == '\t' || *p == ':')) p++;
    if (*p != '\"') return false;
    p++;
    size_t i = 0;
    while (*p && *p != '\"' && i + 1 < out_sz) {
        if (*p == '\\' && *(p + 1)) {
            p++;
            if (*p == 'n') out[i++] = ' ';
            else out[i++] = *p;
        } else {
            out[i++] = (*p == ',') ? ' ' : *p;
        }
        p++;
    }
    out[i] = '\0';
    return true;
}

static bool json_get_double(const char *json, const char *key, double *out) {
    if (!json || !key || !out) return false;
    char pat[128];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *p = strstr(json, pat);
    if (!p) return false;
    p += strlen(pat);
    while (*p && (*p == ' ' || *p == '\t' || *p == ':' || *p == '\"')) p++;
    char *endp = NULL;
    double v = strtod(p, &endp);
    if (endp == p) return false;
    *out = v;
    return true;
}

static bool json_get_int(const char *json, const char *key, int *out) {
    double v = 0;
    if (!json_get_double(json, key, &v)) return false;
    *out = (int)v;
    return true;
}

static int ci_contains(const char *hay, const char *needle) {
    if (!needle || !*needle) return 1;
    if (!hay) return 0;
    size_t nlen = strlen(needle);
    for (const char *p = hay; *p; p++) {
        size_t i = 0;
        while (i < nlen && p[i] && tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) {
            i++;
        }
        if (i == nlen) return 1;
    }
    return 0;
}

/* =========================================================================
 * LIFECYCLE
 * ========================================================================= */

API_EXPORT int engine_init(const char *work_dir) {
    if (work_dir && *work_dir) {
#ifdef _WIN32
        _chdir(work_dir);
#endif
    }
    if (g_initialized) {
        free_inventory(&g_inv);
        g_initialized = false;
    }
    init_inventory(&g_inv);
    load_inventory(&g_inv, "inventory.csv");
    load_budgets(&g_inv, "budgets.csv");
    load_logs(&g_inv, "audit.log");
    load_graph_edges(&g_inv, "graph_edges.csv");
    g_initialized = true;
    log_activity(&g_inv, "C99 Engine initialized with %d items.", g_inv.count);
    jb_autosave();
    return 1;
}

API_EXPORT void engine_shutdown(void) {
    if (!g_initialized) return;
    jb_autosave();
    free_inventory(&g_inv);
    g_initialized = false;
}

API_EXPORT void engine_free_str(char *s) {
    free(s);
}

/* =========================================================================
 * DASHBOARD & INVENTORY API
 * ========================================================================= */

static void append_item_json(JsonBuf *jb, const Item *it, Date today) {
    char p_date[16], m_date[16], e_date[16];
    format_date(it->purchase_date, p_date, sizeof(p_date));
    format_date(it->mfg_date, m_date, sizeof(m_date));
    format_date(it->expiry_date, e_date, sizeof(e_date));
    long days = get_days_remaining(it, today);
    AlertCategory alert = get_alert_category(it, today);

    Date dep_date;
    long dep_days = 0;
    bool has_dep = calculate_depletion_date(it, today, &dep_date, &dep_days);
    char dep_str[16] = "";
    bool spoils_before_use = false;
    if (has_dep) {
        format_date(dep_date, dep_str, sizeof(dep_str));
        spoils_before_use = (compare_dates(dep_date, it->expiry_date) > 0);
    }

    jb_append(jb, "{");
    jb_append(jb, "\"id\":"); jb_append_json_str(jb, it->id);
    jb_append(jb, ",\"name\":"); jb_append_json_str(jb, it->name);
    jb_append(jb, ",\"category\":"); jb_append_json_str(jb, it->category);
    jb_append(jb, ",\"type\":"); jb_append_json_str(jb, get_item_type_str(it->type));
    jb_append(jb, ",\"unit\":"); jb_append_json_str(jb, get_unit_type_str(it->unit));
    jb_append(jb, ",\"purchase_date\":"); jb_append_json_str(jb, p_date);
    jb_append(jb, ",\"mfg_date\":"); jb_append_json_str(jb, m_date);
    jb_append(jb, ",\"expiry_date\":"); jb_append_json_str(jb, e_date);
    jb_appendf(jb, ",\"shelf_life_val\":%d", it->shelf_life_val);
    jb_append(jb, ",\"shelf_life_unit\":"); jb_append_json_str(jb, it->shelf_life_unit);
    jb_appendf(jb, ",\"qty_purchased\":%.4f,\"qty_remaining\":%.4f,\"price_per_unit\":%.2f,\"selling_price\":%.2f",
               it->qty_purchased, it->qty_remaining, it->price_per_unit, it->selling_price);
    jb_appendf(jb, ",\"total_cost\":%.2f,\"qty_consumed\":%.4f,\"qty_wasted\":%.4f,\"qty_sold\":%.4f",
               it->total_cost, it->qty_consumed, it->qty_wasted, it->qty_sold);
    jb_appendf(jb, ",\"money_consumed\":%.2f,\"money_wasted\":%.2f,\"cogs\":%.2f,\"net_revenue\":%.2f,\"stock_value\":%.2f",
               it->money_consumed, it->money_wasted, it->cogs, it->net_revenue, it->qty_remaining * it->price_per_unit);
    long days_held = days_between(it->purchase_date, today);
    if (days_held < 1) days_held = 1;
    double used_qty = it->qty_consumed + it->qty_sold;
    double burn_rate = used_qty / (double)days_held;
    double days_cover = burn_rate > 0.0001 ? (it->qty_remaining / burn_rate) : -1.0;
    bool is_dead = (days_held > 14 && used_qty <= 0.0001 && it->qty_remaining > 0 && alert != ALERT_EXPIRED);
    jb_appendf(jb, ",\"burn_rate\":%.4f,\"days_of_cover\":%.1f,\"is_dead_stock\":%s",
               burn_rate, days_cover, is_dead ? "true" : "false");
    jb_appendf(jb, ",\"days_left\":%ld", days);
    jb_append(jb, ",\"status\":"); jb_append_json_str(jb, get_alert_str(alert));
    jb_appendf(jb, ",\"is_favorite\":%s", it->is_favorite ? "true" : "false");
    jb_append(jb, ",\"notes\":"); jb_append_json_str(jb, it->notes);
    jb_appendf(jb, ",\"has_depletion\":%s,\"depletion_date\":", has_dep ? "true" : "false");
    jb_append_json_str(jb, dep_str);
    jb_appendf(jb, ",\"depletion_days\":%ld,\"spoils_before_use\":%s", dep_days, spoils_before_use ? "true" : "false");
    jb_append(jb, "}");
}

API_EXPORT char *engine_get_dashboard_json(void) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    Date today = get_current_date();
    DashboardStats stats = calculate_dashboard_stats(&g_inv, today);

    JsonBuf jb;
    jb_init(&jb);
    jb_append(&jb, "{\"ok\":true");
    jb_appendf(&jb, ",\"item_count\":%d", g_inv.count);
    jb_appendf(&jb, ",\"total_value\":%.2f,\"net_stock_value_retail\":%.2f,\"total_spent\":%.2f,\"net_revenue\":%.2f,\"cogs\":%.2f,\"total_consumed\":%.2f,\"total_amount_used\":%.2f,\"total_wasted\":%.2f,\"at_risk_value\":%.2f,\"wastage_pct\":%.2f,\"gross_profit\":%.2f,\"net_operating_profit\":%.2f,\"gross_margin_pct\":%.2f,\"net_margin_pct\":%.2f",
               stats.total_value, stats.net_stock_value_retail, stats.total_spent, stats.net_revenue,
               stats.cogs, stats.total_consumed, stats.total_amount_used, stats.total_wasted,
               stats.at_risk_value, stats.wastage_pct, stats.gross_profit, stats.net_operating_profit,
               stats.gross_margin_pct, stats.net_margin_pct);
    jb_appendf(&jb, ",\"expired_count\":%d,\"critical_count\":%d,\"warning_count\":%d,\"near_expiry_count\":%d,\"safe_count\":%d,\"low_stock_count\":%d,\"dead_stock_count\":%d",
               stats.expired_count, stats.critical_count, stats.warning_count, stats.near_expiry_count, stats.safe_count, stats.low_stock_count, stats.dead_stock_count);
    jb_appendf(&jb, ",\"encryption_enabled\":%s", g_inv.encryption_enabled ? "true" : "false");
    jb_appendf(&jb, ",\"undo_depth\":%d,\"redo_depth\":%d",
               g_inv.undo_stack ? g_inv.undo_stack->size : 0,
               g_inv.redo_stack ? g_inv.redo_stack->size : 0);
    jb_appendf(&jb, ",\"hash_buckets\":%d,\"hash_collisions\":%d",
               CHAIN_HASH_BUCKETS, g_inv.id_hash ? g_inv.id_hash->collision_count : 0);
    jb_append(&jb, ",\"splay_root\":");
    jb_append_json_str(&jb, g_inv.access_cache ? g_inv.access_cache->name : "None");

    /* Top 5 FEFO via Min-Heap */
    HeapEntry fefo[8];
    int fefo_n = get_top_k_fefo(&g_inv, 6, today, fefo);
    jb_append(&jb, ",\"fefo_top\":[");
    int fefo_emitted = 0;
    for (int i = 0; i < fefo_n; i++) {
        const Item *it = &g_inv.items[fefo[i].item_idx];
        if (it->qty_remaining <= 1e-6) continue;
        if (fefo_emitted > 0) jb_append(&jb, ",");
        fefo_emitted++;
        jb_append(&jb, "{\"id\":"); jb_append_json_str(&jb, it->id);
        jb_append(&jb, ",\"name\":"); jb_append_json_str(&jb, it->name);
        jb_append(&jb, ",\"category\":"); jb_append_json_str(&jb, it->category);
        jb_appendf(&jb, ",\"days_left\":%ld,\"qty_remaining\":%.2f,\"selling_price\":%.2f,\"unit\":",
                   fefo[i].days_left, it->qty_remaining, it->selling_price);
        jb_append_json_str(&jb, get_unit_type_str(it->unit));
        jb_append(&jb, ",\"status\":"); jb_append_json_str(&jb, get_alert_str(get_alert_category(it, today)));
        jb_append(&jb, "}");
    }
    jb_append(&jb, "]");

    /* Top 5 Wasted via Max-Heap */
    HeapEntry wasted[8];
    int waste_n = get_top_k_wasted(&g_inv, 6, today, wasted);
    jb_append(&jb, ",\"top_wasted\":[");
    int w_out = 0;
    for (int i = 0; i < waste_n; i++) {
        if (wasted[i].key <= 0.0) continue;
        if (w_out > 0) jb_append(&jb, ",");
        jb_append(&jb, "{\"id\":"); jb_append_json_str(&jb, wasted[i].id);
        jb_append(&jb, ",\"name\":"); jb_append_json_str(&jb, wasted[i].name);
        jb_appendf(&jb, ",\"waste_value\":%.2f}", wasted[i].key);
        w_out++;
    }
    jb_append(&jb, "]");

    /* Top 5 Expensive via Max-Heap */
    HeapEntry exp_arr[8];
    int exp_n = get_top_k_expensive(&g_inv, 6, exp_arr);
    jb_append(&jb, ",\"top_expensive\":[");
    for (int i = 0; i < exp_n; i++) {
        if (i > 0) jb_append(&jb, ",");
        jb_append(&jb, "{\"id\":"); jb_append_json_str(&jb, exp_arr[i].id);
        jb_append(&jb, ",\"name\":"); jb_append_json_str(&jb, exp_arr[i].name);
        jb_appendf(&jb, ",\"total_cost\":%.2f}", exp_arr[i].key);
    }
    jb_append(&jb, "]");

    /* Top 5 Profitable via Max-Heap */
    HeapEntry prof_arr[8];
    int prof_n = get_top_k_profitable(&g_inv, 5, today, prof_arr);
    jb_append(&jb, ",\"top_profitable\":[");
    for (int i = 0; i < prof_n; i++) {
        if (i > 0) jb_append(&jb, ",");
        jb_append(&jb, "{\"id\":"); jb_append_json_str(&jb, prof_arr[i].id);
        jb_append(&jb, ",\"name\":"); jb_append_json_str(&jb, prof_arr[i].name);
        jb_appendf(&jb, ",\"net_profit\":%.2f}", prof_arr[i].key);
    }
    jb_append(&jb, "]");

    /* Restock Priority Deque */
    jb_append(&jb, ",\"restock_deque\":[");
    if (g_inv.restock_deque) {
        DequeNode *dn = g_inv.restock_deque->front;
        int dk = 0;
        while (dn && dk < 6) {
            if (dk++ > 0) jb_append(&jb, ",");
            jb_append(&jb, "{\"id\":"); jb_append_json_str(&jb, dn->id);
            jb_append(&jb, ",\"name\":"); jb_append_json_str(&jb, dn->name);
            jb_appendf(&jb, ",\"urgent\":%s}", dn->priority_tag ? "true" : "false");
            dn = dn->next;
        }
    }
    jb_append(&jb, "]");

    /* Category Budgets */
    jb_append(&jb, ",\"budgets\":[");
    for (int i = 0; i < g_inv.budget_count; i++) {
        if (i > 0) jb_append(&jb, ",");
        const CategoryBudget *b = &g_inv.budgets[i];
        jb_append(&jb, "{\"category\":"); jb_append_json_str(&jb, b->category);
        jb_appendf(&jb, ",\"limit\":%.2f,\"spent\":%.2f}", b->budget_limit, b->spent_amount);
    }
    jb_append(&jb, "]");

    /* Monthly Spending */
    double monthly[12];
    analyze_monthly_spending(&g_inv, today.year, monthly);
    jb_append(&jb, ",\"monthly_spending\":[");
    for (int i = 0; i < 12; i++) {
        if (i > 0) jb_append(&jb, ",");
        jb_appendf(&jb, "%.2f", monthly[i]);
    }
    jb_append(&jb, "]");

    /* Category Spending & Wastage */
    double cat_spend[50], cat_waste[50];
    char cats[50][MAX_CATEGORY_LEN];
    int num_cats = 0;
    analyze_categories(&g_inv, cat_spend, cat_waste, cats, &num_cats);
    jb_append(&jb, ",\"category_analytics\":[");
    for (int i = 0; i < num_cats; i++) {
        if (i > 0) jb_append(&jb, ",");
        jb_append(&jb, "{\"category\":"); jb_append_json_str(&jb, cats[i]);
        jb_appendf(&jb, ",\"spent\":%.2f,\"wasted\":%.2f}", cat_spend[i], cat_waste[i]);
    }
    jb_append(&jb, "]}");
    return jb.buf;
}

API_EXPORT char *engine_get_inventory_json(const char *query, const char *status_filter, const char *sort_field, int ascending, const char *sort_algo) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    Date today = get_current_date();

    const char *sfield = (sort_field && *sort_field) ? sort_field : "ExpiryDate";
    if (sort_algo && strcmp(sort_algo, "mergesort") == 0) {
        sort_inventory_mergesort(&g_inv, sfield, ascending != 0);
    } else {
        sort_inventory(&g_inv, sfield, ascending != 0);
    }

    int expired_cnt = 0, critical_cnt = 0, warning_cnt = 0, safe_cnt = 0, fav_cnt = 0;
    for (int i = 0; i < g_inv.count; i++) {
        if (g_inv.items[i].is_favorite) fav_cnt++;
        AlertCategory ac = get_alert_category(&g_inv.items[i], today);
        if (ac == ALERT_EXPIRED) expired_cnt++;
        else if (ac == ALERT_CRITICAL) critical_cnt++;
        else if (ac == ALERT_WARNING) warning_cnt++;
        else safe_cnt++;
    }

    JsonBuf jb;
    jb_init(&jb);
    jb_append(&jb, "{\"ok\":true");
    jb_appendf(&jb, ",\"counts\":{\"all\":%d,\"expired\":%d,\"critical\":%d,\"warning\":%d,\"safe\":%d,\"favorites\":%d}",
               g_inv.count, expired_cnt, critical_cnt, warning_cnt, safe_cnt, fav_cnt);
    jb_append(&jb, ",\"items\":[");

    int emitted = 0;
    for (int i = 0; i < g_inv.count; i++) {
        const Item *it = &g_inv.items[i];
        if (it->qty_remaining <= 1e-6) continue;
        if (query && *query) {
            if (!ci_contains(it->name, query) && !ci_contains(it->category, query) && !ci_contains(it->id, query)) {
                continue;
            }
        }
        const char *st = get_alert_str(get_alert_category(it, today));
        if (status_filter && *status_filter && strcmp(status_filter, "All") != 0) {
            if (strcmp(status_filter, "Favorites") == 0) {
                if (!it->is_favorite) continue;
            } else if (strcmp(status_filter, st) != 0) {
                continue;
            }
        }
        if (emitted > 0) jb_append(&jb, ",");
        append_item_json(&jb, it, today);
        emitted++;
    }
    jb_append(&jb, "]}");
    return jb.buf;
}

API_EXPORT char *engine_autocomplete_json(const char *prefix) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    char ids[12][ID_LEN];
    char names[12][MAX_NAME_LEN];
    char cats[12][MAX_CATEGORY_LEN];
    int n = trie_autocomplete(g_inv.name_trie, prefix ? prefix : "", ids, names, cats, 12);

    JsonBuf jb;
    jb_init(&jb);
    jb_append(&jb, "{\"ok\":true,\"matches\":[");
    for (int i = 0; i < n; i++) {
        if (i > 0) jb_append(&jb, ",");
        jb_append(&jb, "{\"id\":"); jb_append_json_str(&jb, ids[i]);
        jb_append(&jb, ",\"name\":"); jb_append_json_str(&jb, names[i]);
        jb_append(&jb, ",\"category\":"); jb_append_json_str(&jb, cats[i]);
        jb_append(&jb, "}");
    }
    jb_append(&jb, "]}");
    return jb.buf;
}

API_EXPORT char *engine_get_item_detail_json(const char *id) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    int steps = 0;
    int idx = g_inv.id_hash ? cht_get(g_inv.id_hash, id, &steps) : find_item_index(&g_inv, id);
    if (idx < 0 || idx >= g_inv.count) return jb_status_json(false, "Item ID not found");

    bool splay_hit = false;
    access_item_in_cache(&g_inv, id, &splay_hit);
    Date today = get_current_date();

    JsonBuf jb;
    jb_init(&jb);
    jb_append(&jb, "{\"ok\":true,\"hash_steps\":");
    jb_appendf(&jb, "%d,\"splay_hit\":%s,\"item\":", steps, splay_hit ? "true" : "false");
    append_item_json(&jb, &g_inv.items[idx], today);

    /* Paired graph neighbors */
    jb_append(&jb, ",\"neighbors\":[");
    if (g_inv.pairing_graph) {
        int v = graph_find_vertex(g_inv.pairing_graph, id);
        if (v != -1) {
            GraphAdjNode *cur = g_inv.pairing_graph->adj_list[v];
            int k = 0;
            while (cur) {
                if (k > 0) jb_append(&jb, ",");
                const GraphVertex *nv = &g_inv.pairing_graph->vertices[cur->dest];
                jb_append(&jb, "{\"id\":"); jb_append_json_str(&jb, nv->id);
                jb_append(&jb, ",\"name\":"); jb_append_json_str(&jb, nv->name);
                jb_append(&jb, ",\"relation\":"); jb_append_json_str(&jb, cur->relation);
                jb_append(&jb, "}");
                k++;
                cur = cur->next;
            }
        }
    }
    jb_append(&jb, "]}");
    return jb.buf;
}

static bool populate_item_from_json(const char *json, Item *item, bool is_new, char *err, size_t err_sz) {
    char name[MAX_NAME_LEN] = "";
    char cat[MAX_CATEGORY_LEN] = "General";
    char type_s[16] = "Solid";
    char unit_s[16] = "kg";
    char pdate_s[16] = "";
    char mdate_s[16] = "";
    char sl_unit[16] = "Days";
    char notes[MAX_NOTES_LEN] = "";
    int sl_val = 30;
    double qty_p = 1.0, price = 0.0, sell_price = 0.0;
    int fav = 0;

    if (!json_get_str(json, "name", name, sizeof(name)) || strlen(name) == 0) {
        snprintf(err, err_sz, "Item Name cannot be empty.");
        return false;
    }
    json_get_str(json, "category", cat, sizeof(cat));
    if (strlen(cat) == 0) strcpy(cat, "General");
    json_get_str(json, "type", type_s, sizeof(type_s));
    json_get_str(json, "unit", unit_s, sizeof(unit_s));
    json_get_str(json, "purchase_date", pdate_s, sizeof(pdate_s));
    json_get_str(json, "mfg_date", mdate_s, sizeof(mdate_s));
    json_get_int(json, "shelf_life_val", &sl_val);
    json_get_str(json, "shelf_life_unit", sl_unit, sizeof(sl_unit));
    json_get_double(json, "qty_purchased", &qty_p);
    json_get_double(json, "price_per_unit", &price);
    json_get_double(json, "selling_price", &sell_price);
    json_get_str(json, "notes", notes, sizeof(notes));
    json_get_int(json, "is_favorite", &fav);

    Date today = get_current_date();
    Date pd = today;
    if (strlen(pdate_s) > 0 && !parse_date(pdate_s, &pd)) {
        snprintf(err, err_sz, "Invalid Purchase Date (use YYYY-MM-DD).");
        return false;
    }
    Date md = pd;
    if (strlen(mdate_s) > 0 && !parse_date(mdate_s, &md)) {
        snprintf(err, err_sz, "Invalid Mfg Date (use YYYY-MM-DD).");
        return false;
    }
    if (sl_val <= 0 || qty_p <= 0 || price < 0) {
        snprintf(err, err_sz, "Shelf life and quantity must be positive, price non-negative.");
        return false;
    }

    ItemType itype = TYPE_SOLID;
    UnitType u = UNIT_KG;
    parse_item_type(type_s, &itype);
    parse_unit_type(unit_s, &u);

    if (is_new) {
        memset(item, 0, sizeof(Item));
        generate_unique_id(&g_inv, item->id, sizeof(item->id));
        item->qty_remaining = qty_p;
    } else {
        double diff = qty_p - item->qty_purchased;
        double new_rem = item->qty_remaining + diff;
        if (new_rem < 0) new_rem = 0;
        item->qty_remaining = new_rem;
    }

    strncpy(item->name, name, MAX_NAME_LEN - 1);
    strncpy(item->category, cat, MAX_CATEGORY_LEN - 1);
    item->type = itype;
    item->unit = u;
    item->purchase_date = pd;
    item->mfg_date = md;
    item->shelf_life_val = sl_val;
    strncpy(item->shelf_life_unit, sl_unit, sizeof(item->shelf_life_unit) - 1);
    item->expiry_date = add_shelf_life(md, sl_val, item->shelf_life_unit);
    item->qty_purchased = qty_p;
    item->price_per_unit = price;
    item->selling_price = (sell_price > 0) ? sell_price : (price * 1.20);
    strncpy(item->notes, notes, MAX_NOTES_LEN - 1);
    item->is_favorite = fav ? 1 : 0;
    recalculate_item_financials(item);
    return true;
}

API_EXPORT char *engine_add_item_json(const char *json_payload, int allow_duplicate) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    Item item;
    char err[128] = "";
    if (!populate_item_from_json(json_payload, &item, true, err, sizeof(err))) {
        return jb_status_json(false, err);
    }
    if (!allow_duplicate && detect_duplicate_item(&g_inv, item.name) != -1) {
        JsonBuf jb;
        jb_init(&jb);
        jb_append(&jb, "{\"ok\":false,\"duplicate\":true,\"message\":");
        char msg[160];
        snprintf(msg, sizeof(msg), "Item '%s' already exists. Confirm duplicate add?", item.name);
        jb_append_json_str(&jb, msg);
        jb_append(&jb, "}");
        return jb.buf;
    }
    if (!add_item(&g_inv, item)) return jb_status_json(false, "Memory allocation failed");
    jb_autosave();
    char msg[128];
    snprintf(msg, sizeof(msg), "Added %s (%s) via C99 Engine.", item.name, item.id);
    return jb_status_json(true, msg);
}

API_EXPORT char *engine_edit_item_json(const char *id, const char *json_payload) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    int idx = find_item_index(&g_inv, id);
    if (idx == -1) return jb_status_json(false, "Item ID not found");
    Item item = g_inv.items[idx];
    char err[128] = "";
    if (!populate_item_from_json(json_payload, &item, false, err, sizeof(err))) {
        return jb_status_json(false, err);
    }
    if (!edit_item(&g_inv, id, item)) return jb_status_json(false, "Failed to update item");
    jb_autosave();
    return jb_status_json(true, "Item updated in C99 Engine.");
}

API_EXPORT char *engine_delete_item_json(const char *id) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    if (!delete_item(&g_inv, id)) return jb_status_json(false, "Item ID not found");
    jb_autosave();
    return jb_status_json(true, "Item deleted & pushed onto C Undo Stack.");
}

API_EXPORT char *engine_consume_item_json(const char *id, double qty) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    if (!record_item_consumption(&g_inv, id, qty)) {
        return jb_status_json(false, "Invalid consumption quantity or item not found.");
    }
    jb_autosave();

    int idx = find_item_index(&g_inv, id);
    Date today = get_current_date();
    Date dep;
    long d_left = 0;
    char msg[256];
    if (idx != -1 && calculate_depletion_date(&g_inv.items[idx], today, &dep, &d_left)) {
        char dep_s[16], exp_s[16];
        format_date(dep, dep_s, sizeof(dep_s));
        format_date(g_inv.items[idx].expiry_date, exp_s, sizeof(exp_s));
        if (compare_dates(dep, g_inv.items[idx].expiry_date) > 0) {
            snprintf(msg, sizeof(msg), "Consumption logged. Warning: predicted depletion (%s) is AFTER expiry (%s)!", dep_s, exp_s);
        } else {
            snprintf(msg, sizeof(msg), "Consumption logged. Predicted depletion (%s) is before expiry (%s).", dep_s, exp_s);
        }
    } else {
        snprintf(msg, sizeof(msg), "Consumption logged in C99 Engine.");
    }
    return jb_status_json(true, msg);
}

API_EXPORT char *engine_dispatch_item_json(const char *id, double qty) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    if (!record_item_dispatch(&g_inv, id, qty)) {
        return jb_status_json(false, "Invalid dispatch quantity or item not found.");
    }
    jb_autosave();
    return jb_status_json(true, "Dispatch logged in C99 Engine.");
}

API_EXPORT char *engine_waste_item_json(const char *id, double qty) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    if (!record_item_waste(&g_inv, id, qty)) {
        return jb_status_json(false, "Invalid waste quantity or item not found.");
    }
    jb_autosave();
    return jb_status_json(true, "Waste recorded in C99 Engine.");
}

API_EXPORT char *engine_sell_item_json(const char *id, double qty, double discount) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    int idx = find_item_index(&g_inv, id);
    if (idx == -1) return jb_status_json(false, "Item not found.");
    if (get_alert_category(&g_inv.items[idx], get_current_date()) == ALERT_EXPIRED) {
        return jb_status_json(false, "Cannot sell expired product! Please dispose of it.");
    }
    if (!record_item_sale(&g_inv, id, qty, discount)) {
        return jb_status_json(false, "Invalid sale quantity.");
    }
    jb_autosave();
    char msg[160];
    snprintf(msg, sizeof(msg), "Sold %.2f %s of %s.", qty, get_unit_type_str(g_inv.items[idx].unit), g_inv.items[idx].name);
    return jb_status_json(true, msg);
}

API_EXPORT char *engine_restock_item_json(const char *id, double add_qty, double new_cost_price) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    if (!record_item_restock(&g_inv, id, add_qty, new_cost_price)) {
        return jb_status_json(false, "Invalid restock quantity or item not found.");
    }
    jb_autosave();
    return jb_status_json(true, "Stock replenished in C99 Engine.");
}

API_EXPORT char *engine_import_csv_json(const char *csv_text) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    if (!csv_text || !*csv_text) return jb_status_json(false, "Empty CSV input.");

    char *copy = (char *)malloc(strlen(csv_text) + 1);
    if (!copy) return jb_status_json(false, "Memory allocation failed.");
    strcpy(copy, csv_text);

    Date today = get_current_date();
    int imported = 0, skipped = 0;
    char *line = strtok(copy, "\r\n");
    while (line) {
        if (strlen(line) > 0 && strncmp(line, "Name,", 5) != 0 && strncmp(line, "name,", 5) != 0) {
            /* Format: Name,Category,Type,Unit,ShelfLifeVal,ShelfLifeUnit,Qty,CostPrice,SellingPrice,Notes */
            char *cols[10] = {0};
            int c = 0;
            char *p = line;
            while (c < 10 && p) {
                cols[c++] = p;
                char *comma = strchr(p, ',');
                if (comma) { *comma = '\0'; p = comma + 1; }
                else p = NULL;
            }
            if (c >= 8 && strlen(cols[0]) > 0) {
                Item it;
                memset(&it, 0, sizeof(Item));
                generate_unique_id(&g_inv, it.id, sizeof(it.id));
                snprintf(it.name, MAX_NAME_LEN, "%s", cols[0]);
                snprintf(it.category, MAX_CATEGORY_LEN, "%s", strlen(cols[1]) ? cols[1] : "Grocery");
                it.type = TYPE_PIECE;
                parse_item_type(cols[2], &it.type);
                it.unit = UNIT_PIECE;
                parse_unit_type(cols[3], &it.unit);
                it.purchase_date = today;
                it.mfg_date = today;
                it.shelf_life_val = atoi(cols[4]) > 0 ? atoi(cols[4]) : 30;
                snprintf(it.shelf_life_unit, sizeof(it.shelf_life_unit), "%s", strlen(cols[5]) ? cols[5] : "Days");
                it.expiry_date = add_shelf_life(it.mfg_date, it.shelf_life_val, it.shelf_life_unit);
                it.qty_purchased = atof(cols[6]) > 0 ? atof(cols[6]) : 1.0;
                it.qty_remaining = it.qty_purchased;
                it.price_per_unit = atof(cols[7]) >= 0 ? atof(cols[7]) : 0.0;
                it.selling_price = (c >= 9 && atof(cols[8]) > 0) ? atof(cols[8]) : (it.price_per_unit * 1.20);
                if (c >= 10 && cols[9]) snprintf(it.notes, MAX_NOTES_LEN, "%s", cols[9]);
                if (add_item(&g_inv, it)) imported++;
                else skipped++;
            } else {
                skipped++;
            }
        }
        line = strtok(NULL, "\r\n");
    }
    free(copy);
    jb_autosave();
    char msg[128];
    snprintf(msg, sizeof(msg), "Imported %d item(s) (%d skipped).", imported, skipped);
    return jb_status_json(imported > 0, msg);
}

API_EXPORT char *engine_toggle_favorite_json(const char *id) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    if (!toggle_favorite(&g_inv, id)) return jb_status_json(false, "Item not found");
    jb_autosave();
    return jb_status_json(true, "Favorite toggled.");
}

API_EXPORT char *engine_undo_json(void) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    if (!undo_last_operation(&g_inv)) return jb_status_json(false, "Undo stack is empty.");
    jb_autosave();
    return jb_status_json(true, "Undid last operation via C Linked Undo Stack.");
}

API_EXPORT char *engine_redo_json(void) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    if (!redo_last_operation(&g_inv)) return jb_status_json(false, "Redo stack is empty.");
    jb_autosave();
    return jb_status_json(true, "Redid operation via C Linked Redo Stack.");
}

API_EXPORT char *engine_get_logs_json(void) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    ActivityLog ordered[MAX_LOGS];
    int n = g_inv.log_queue ? clog_get_chronological(g_inv.log_queue, ordered, MAX_LOGS) : g_inv.log_count;

    JsonBuf jb;
    jb_init(&jb);
    jb_append(&jb, "{\"ok\":true");
    if (g_inv.log_queue) {
        jb_appendf(&jb, ",\"queue_meta\":{\"front\":%d,\"rear\":%d,\"count\":%d,\"capacity\":%d,\"total_enqueued\":%ld}",
                   g_inv.log_queue->front, g_inv.log_queue->rear, g_inv.log_queue->count,
                   g_inv.log_queue->capacity, g_inv.log_queue->total_enqueued);
    }
    jb_append(&jb, ",\"logs\":[");
    for (int i = n - 1; i >= 0; i--) {
        if (i < n - 1) jb_append(&jb, ",");
        jb_append(&jb, "{\"timestamp\":"); jb_append_json_str(&jb, ordered[i].timestamp);
        jb_append(&jb, ",\"description\":"); jb_append_json_str(&jb, ordered[i].description);
        jb_append(&jb, "}");
    }
    jb_append(&jb, "]}");
    return jb.buf;
}

API_EXPORT char *engine_set_budget_json(const char *category, double limit) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    if (!category || !*category || limit < 0) return jb_status_json(false, "Invalid category or budget limit.");
    set_category_budget(&g_inv, category, limit);
    jb_autosave();
    return jb_status_json(true, "Budget limit updated.");
}

API_EXPORT char *engine_toggle_encryption_json(void) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    g_inv.encryption_enabled = !g_inv.encryption_enabled;
    log_activity(&g_inv, "Toggled XOR encryption to %s", g_inv.encryption_enabled ? "ENABLED" : "DISABLED");
    jb_autosave();
    return jb_status_json(true, g_inv.encryption_enabled ? "XOR Encryption ENABLED (0x5A)." : "XOR Encryption DISABLED.");
}

API_EXPORT char *engine_backup_json(void) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    if (!create_backup(&g_inv)) return jb_status_json(false, "Failed to create backup files.");
    return jb_status_json(true, "Backup (.bak) created by C Engine.");
}

API_EXPORT char *engine_restore_json(void) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    if (!restore_from_backup(&g_inv)) return jb_status_json(false, "Failed to restore from .bak files.");
    return jb_status_json(true, "Restored active databases from backup.");
}

API_EXPORT char *engine_export_report_json(const char *filepath) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    const char *p = (filepath && *filepath) ? filepath : "inventory_report.csv";
    if (!export_inventory_report(&g_inv, p, get_current_date())) {
        return jb_status_json(false, "Failed to export CSV report.");
    }
    char msg[256];
    snprintf(msg, sizeof(msg), "Report exported to %s", p);
    return jb_status_json(true, msg);
}

API_EXPORT char *engine_export_bill_json(const char *filepath, const char *status_filter) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    const char *p = (filepath && *filepath) ? filepath : "Project_Bill.md";
    if (!export_inventory_bill_md(&g_inv, p, status_filter ? status_filter : "All", get_current_date())) {
        return jb_status_json(false, "Failed to export Markdown bill.");
    }
    char msg[256];
    snprintf(msg, sizeof(msg), "Bill saved to %s", p);
    return jb_status_json(true, msg);
}

/* =========================================================================
 * CS233AI DATA STRUCTURES EXPLORER APIS (LIVE ON INVENTORY)
 * ========================================================================= */

API_EXPORT char *engine_ds_linear_json(const char *op, const char *arg) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    Date today = get_current_date();
    JsonBuf jb;
    jb_init(&jb);

    if (op && strcmp(op, "sll_cycle_test") == 0) {
        SinglyLinkedList *sll = sll_create();
        int lim = g_inv.count < 8 ? g_inv.count : 8;
        for (int i = 0; i < lim; i++) {
            sll_push_back(sll, g_inv.items[i].id, g_inv.items[i].name, get_days_remaining(&g_inv.items[i], today));
        }
        bool inject = (arg && strcmp(arg, "inject_cycle") == 0 && sll->size >= 2);
        SLLNode *tail = sll->head;
        SLLNode *target = sll->head ? sll->head->next : NULL;
        if (inject && tail && target) {
            while (tail->next) tail = tail->next;
            tail->next = target;
        }
        char loop_id[ID_LEN] = "";
        bool has_cycle = sll_detect_cycle(sll, loop_id, sizeof(loop_id));
        if (inject && tail) tail->next = NULL; /* Clean cycle before freeing */

        jb_append(&jb, "{\"ok\":true,\"op\":\"sll_cycle_test\"");
        jb_appendf(&jb, ",\"has_cycle\":%s,\"loop_entry_id\":", has_cycle ? "true" : "false");
        jb_append_json_str(&jb, loop_id);
        jb_append(&jb, ",\"nodes\":[");
        SLLNode *cur = sll->head;
        int idx = 0;
        while (cur) {
            if (idx > 0) jb_append(&jb, ",");
            jb_append(&jb, "{\"id\":"); jb_append_json_str(&jb, cur->id);
            jb_append(&jb, ",\"name\":"); jb_append_json_str(&jb, cur->name);
            jb_appendf(&jb, ",\"days_left\":%ld}", cur->days_left);
            cur = cur->next;
            idx++;
        }
        jb_append(&jb, "]}");
        sll_free(sll);
        return jb.buf;
    }

    if (op && strcmp(op, "cll_josephus") == 0) {
        int step_k = (arg && atoi(arg) >= 1) ? atoi(arg) : 2;
        CircularLinkedList *cll = cll_create();
        for (int i = 0; i < g_inv.count && i < 12; i++) {
            cll_insert(cll, g_inv.items[i].name);
        }
        if (cll->size == 0) {
            cll_insert(cll, "Grocery");
            cll_insert(cll, "Medicine");
            cll_insert(cll, "Cosmetics");
            cll_insert(cll, "Stationery");
        }
        char trace[1024] = "", winner[MAX_NAME_LEN] = "";
        int init_size = cll->size;
        cll_josephus_audit(cll, step_k, trace, sizeof(trace), winner, sizeof(winner));
        jb_append(&jb, "{\"ok\":true,\"op\":\"cll_josephus\"");
        jb_appendf(&jb, ",\"n\":%d,\"k\":%d,\"elimination_order\":", init_size, step_k);
        jb_append_json_str(&jb, trace);
        jb_append(&jb, ",\"final_audit_target\":");
        jb_append_json_str(&jb, winner);
        jb_append(&jb, "}");
        cll_free(cll);
        return jb.buf;
    }

    if (op && strcmp(op, "sparse_matrix") == 0) {
        char cats[MAX_BUDGETS][MAX_CATEGORY_LEN];
        int num_cats = 0;
        SparseMatrix *sm = build_waste_sparse_matrix(&g_inv, today, cats, &num_cats);
        int total_cells = sm->rows * sm->cols;
        double sparsity = total_cells > 0 ? (100.0 * (total_cells - sm->non_zero_count) / total_cells) : 100.0;

        jb_append(&jb, "{\"ok\":true,\"op\":\"sparse_matrix\"");
        jb_appendf(&jb, ",\"rows\":%d,\"cols\":%d,\"non_zero\":%d,\"sparsity_pct\":%.1f",
                   sm->rows, sm->cols, sm->non_zero_count, sparsity);
        jb_append(&jb, ",\"triplets\":[");
        const char *months[] = {"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
        SparseNode *cur = sm->head;
        int k = 0;
        while (cur) {
            if (k > 0) jb_append(&jb, ",");
            jb_appendf(&jb, "{\"row\":%d,\"col\":%d,\"category\":", cur->row, cur->col);
            jb_append_json_str(&jb, cur->row_label);
            jb_append(&jb, ",\"month\":");
            jb_append_json_str(&jb, (cur->col >= 0 && cur->col < 12) ? months[cur->col] : "?");
            jb_appendf(&jb, ",\"waste_value\":%.2f}", cur->value);
            cur = cur->next;
            k++;
        }
        jb_append(&jb, "]}");
        sparse_free(sm);
        return jb.buf;
    }

    /* Default: Doubly Linked List operations */
    DoublyLinkedList *dll = dll_create();
    for (int i = 0; i < g_inv.count; i++) dll_push_back(dll, g_inv.items[i]);

    const char *mode_desc = "Forward Doubly Linked List traversal (head -> tail)";
    if (op && strcmp(op, "dll_reverse_iter") == 0) {
        dll_reverse_iterative(dll);
        mode_desc = "Reversed via Iterative pointer swap (prev <-> next)";
    } else if (op && strcmp(op, "dll_reverse_rec") == 0) {
        dll_reverse_recursive(dll);
        mode_desc = "Reversed via Recursive pointer unwind";
    } else if (op && strcmp(op, "dll_split") == 0) {
        DoublyLinkedList *h1 = dll_create();
        DoublyLinkedList *h2 = dll_create();
        dll_split_halves(dll, h1, h2);
        jb_append(&jb, "{\"ok\":true,\"op\":\"dll_split\"");
        jb_append(&jb, ",\"first_half\":[");
        DLLNode *c = h1->head;
        for (int i = 0; c; i++, c = c->next) {
            if (i > 0) jb_append(&jb, ",");
            jb_append(&jb, "{\"id\":"); jb_append_json_str(&jb, c->data.id);
            jb_append(&jb, ",\"name\":"); jb_append_json_str(&jb, c->data.name);
            jb_append(&jb, "}");
        }
        jb_append(&jb, "],\"second_half\":[");
        c = h2->head;
        for (int i = 0; c; i++, c = c->next) {
            if (i > 0) jb_append(&jb, ",");
            jb_append(&jb, "{\"id\":"); jb_append_json_str(&jb, c->data.id);
            jb_append(&jb, ",\"name\":"); jb_append_json_str(&jb, c->data.name);
            jb_append(&jb, "}");
        }
        jb_append(&jb, "]}");
        dll_free(h1);
        dll_free(h2);
        dll_free(dll);
        return jb.buf;
    }

    jb_append(&jb, "{\"ok\":true,\"op\":\"dll_view\",\"description\":");
    jb_append_json_str(&jb, mode_desc);
    jb_appendf(&jb, ",\"size\":%d,\"nodes\":[", dll->size);
    DLLNode *cur = dll->head;
    int idx = 0;
    while (cur) {
        if (idx > 0) jb_append(&jb, ",");
        jb_append(&jb, "{\"id\":"); jb_append_json_str(&jb, cur->data.id);
        jb_append(&jb, ",\"name\":"); jb_append_json_str(&jb, cur->data.name);
        jb_append(&jb, ",\"category\":"); jb_append_json_str(&jb, cur->data.category);
        jb_appendf(&jb, ",\"days_left\":%ld", get_days_remaining(&cur->data, today));
        jb_append(&jb, ",\"prev_id\":"); jb_append_json_str(&jb, cur->prev ? cur->prev->data.id : "NULL");
        jb_append(&jb, ",\"next_id\":"); jb_append_json_str(&jb, cur->next ? cur->next->data.id : "NULL");
        jb_append(&jb, "}");
        cur = cur->next;
        idx++;
    }
    jb_append(&jb, "]}");
    dll_free(dll);
    return jb.buf;
}

static void jb_append_expr_node(JsonBuf *jb, const ExprTreeNode *n) {
    if (!n) { jb_append(jb, "null"); return; }
    jb_append(jb, "{\"label\":"); jb_append_json_str(jb, n->token);
    jb_appendf(jb, ",\"is_op\":%s,\"left\":", n->is_op ? "true" : "false");
    jb_append_expr_node(jb, n->left);
    jb_append(jb, ",\"right\":");
    jb_append_expr_node(jb, n->right);
    jb_append(jb, "}");
}

API_EXPORT char *engine_ds_stack_queue_json(const char *op, const char *arg) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    JsonBuf jb;
    jb_init(&jb);

    if (op && strcmp(op, "expr_eval") == 0) {
        const char *infix = (arg && *arg) ? arg : "(12 * 65) + (4 * 45) - 50";
        char bal[128] = "", postfix[512] = "", err[128] = "";
        bool balanced = check_balanced_parentheses(infix, bal, sizeof(bal));
        bool converted = balanced && infix_to_postfix(infix, postfix, sizeof(postfix), err, sizeof(err));
        double stack_val = 0.0;
        bool evaluated = converted && evaluate_postfix(postfix, &stack_val, err, sizeof(err));

        ExprTreeNode *etree = converted ? expr_tree_build_from_postfix(postfix) : NULL;
        bool tree_ok = false;
        double tree_val = etree ? expr_tree_eval(etree, &tree_ok) : 0.0;
        char pre[512] = "", ino[512] = "", post[512] = "";
        if (etree) {
            expr_tree_preorder(etree, pre, sizeof(pre));
            expr_tree_inorder(etree, ino, sizeof(ino));
            expr_tree_postorder(etree, post, sizeof(post));
        }

        jb_append(&jb, "{\"ok\":true,\"op\":\"expr_eval\"");
        jb_append(&jb, ",\"infix\":"); jb_append_json_str(&jb, infix);
        jb_appendf(&jb, ",\"balanced\":%s,\"balance_detail\":", balanced ? "true" : "false");
        jb_append_json_str(&jb, bal);
        jb_appendf(&jb, ",\"valid\":%s,\"error\":", (converted && evaluated) ? "true" : "false");
        jb_append_json_str(&jb, err);
        jb_append(&jb, ",\"postfix\":"); jb_append_json_str(&jb, postfix);
        jb_appendf(&jb, ",\"stack_result\":%.4f,\"tree_result\":%.4f", stack_val, tree_val);
        jb_append(&jb, ",\"preorder\":"); jb_append_json_str(&jb, pre);
        jb_append(&jb, ",\"inorder\":"); jb_append_json_str(&jb, ino);
        jb_append(&jb, ",\"postorder\":"); jb_append_json_str(&jb, post);
        jb_append(&jb, ",\"tree\":"); jb_append_expr_node(&jb, etree);
        jb_append(&jb, "}");
        expr_tree_free(etree);
        return jb.buf;
    }

    if (op && strcmp(op, "hanoi") == 0) {
        int disks = (arg && atoi(arg) >= 1) ? atoi(arg) : 3;
        if (disks > 6) disks = 6;
        HanoiMove moves[128];
        int move_count = 0;
        solve_tower_of_hanoi_iterative(disks, 'A', 'C', 'B', moves, 128, &move_count);
        jb_append(&jb, "{\"ok\":true,\"op\":\"hanoi\"");
        jb_appendf(&jb, ",\"disks\":%d,\"move_count\":%d,\"moves\":[", disks, move_count);
        for (int i = 0; i < move_count; i++) {
            if (i > 0) jb_append(&jb, ",");
            jb_appendf(&jb, "{\"step\":%d,\"crate\":%d,\"from\":\"%c\",\"to\":\"%c\"}",
                       i + 1, moves[i].disk, moves[i].from_peg, moves[i].to_peg);
        }
        jb_append(&jb, "]}");
        return jb.buf;
    }

    if (op && strcmp(op, "minmax_stack") == 0) {
        MinMaxStack mm;
        mmstack_init(&mm);
        jb_append(&jb, "{\"ok\":true,\"op\":\"minmax_stack\",\"frames\":[");
        int lim = g_inv.count < 12 ? g_inv.count : 12;
        for (int i = 0; i < lim; i++) {
            mmstack_push(&mm, g_inv.items[i].total_cost);
            double cur_min = 0, cur_max = 0;
            mmstack_get_min(&mm, &cur_min);
            mmstack_get_max(&mm, &cur_max);
            if (i > 0) jb_append(&jb, ",");
            jb_append(&jb, "{\"id\":"); jb_append_json_str(&jb, g_inv.items[i].id);
            jb_append(&jb, ",\"name\":"); jb_append_json_str(&jb, g_inv.items[i].name);
            jb_appendf(&jb, ",\"pushed_cost\":%.2f,\"stack_min\":%.2f,\"stack_max\":%.2f}",
                       g_inv.items[i].total_cost, cur_min, cur_max);
        }
        jb_append(&jb, "]}");
        return jb.buf;
    }

    if (op && strcmp(op, "dual_adapters") == 0) {
        StackViaTwoQueues *s2q = s2q_create();
        QueueViaTwoStacks q2s;
        q2s_init(&q2s);
        int lim = g_inv.count < 6 ? g_inv.count : 6;
        for (int i = 0; i < lim; i++) {
            s2q_push(s2q, i + 1, g_inv.items[i].name);
            q2s_enqueue(&q2s, g_inv.items[i].price_per_unit);
        }
        jb_append(&jb, "{\"ok\":true,\"op\":\"dual_adapters\",\"stack_via_2_queues_pop\":[");
        int val;
        char lbl[MAX_NAME_LEN];
        int k = 0;
        while (s2q_pop(s2q, &val, lbl, sizeof(lbl))) {
            if (k++ > 0) jb_append(&jb, ",");
            jb_append(&jb, "{\"seq\":");
            jb_appendf(&jb, "%d,\"name\":", val);
            jb_append_json_str(&jb, lbl);
            jb_append(&jb, "}");
        }
        jb_append(&jb, "],\"queue_via_2_stacks_deq\":[");
        double dv;
        k = 0;
        while (q2s_dequeue(&q2s, &dv)) {
            if (k++ > 0) jb_append(&jb, ",");
            jb_appendf(&jb, "%.2f", dv);
        }
        jb_append(&jb, "]}");
        s2q_free(s2q);
        return jb.buf;
    }

    /* Deque view / pop */
    if (op && strcmp(op, "deque_pop_front") == 0 && g_inv.restock_deque) {
        char id[ID_LEN] = "", name[MAX_NAME_LEN] = "";
        deque_pop_front(g_inv.restock_deque, id, sizeof(id), name, sizeof(name));
    } else if (op && strcmp(op, "deque_pop_back") == 0 && g_inv.restock_deque) {
        char id[ID_LEN] = "", name[MAX_NAME_LEN] = "";
        deque_pop_back(g_inv.restock_deque, id, sizeof(id), name, sizeof(name));
    } else if (op && strcmp(op, "deque_rebuild") == 0) {
        rebuild_inventory_indices(&g_inv);
    }

    jb_append(&jb, "{\"ok\":true,\"op\":\"deque_view\",\"items\":[");
    if (g_inv.restock_deque) {
        DequeNode *cur = g_inv.restock_deque->front;
        int k = 0;
        while (cur) {
            if (k++ > 0) jb_append(&jb, ",");
            jb_append(&jb, "{\"id\":"); jb_append_json_str(&jb, cur->id);
            jb_append(&jb, ",\"name\":"); jb_append_json_str(&jb, cur->name);
            jb_append(&jb, ",\"priority\":"); jb_append_json_str(&jb, cur->priority_tag ? "URGENT (Front)" : "Routine (Rear)");
            jb_append(&jb, "}");
            cur = cur->next;
        }
    }
    jb_append(&jb, "]}");
    return jb.buf;
}

static void jb_append_bst_node(JsonBuf *jb, const BSTNode *n) {
    if (!n) { jb_append(jb, "null"); return; }
    jb_append(jb, "{\"id\":"); jb_append_json_str(jb, n->id);
    jb_append(jb, ",\"name\":"); jb_append_json_str(jb, n->name);
    jb_appendf(jb, ",\"key\":%ld,\"label\":\"%s (%ldd)\",\"left\":", n->key, n->id, n->key);
    jb_append_bst_node(jb, n->left);
    jb_append(jb, ",\"right\":");
    jb_append_bst_node(jb, n->right);
    jb_append(jb, "}");
}

static void jb_append_avl_node(JsonBuf *jb, const AVLNode *n) {
    if (!n) { jb_append(jb, "null"); return; }
    int bf = avl_balance_factor(n);
    jb_append(jb, "{\"id\":"); jb_append_json_str(jb, n->id);
    jb_append(jb, ",\"name\":"); jb_append_json_str(jb, n->name);
    jb_appendf(jb, ",\"key\":%ld,\"bf\":%d,\"height\":%d,\"label\":\"%s (bf=%d)\",\"left\":",
               n->key, bf, n->height, n->id, bf);
    jb_append_avl_node(jb, n->left);
    jb_append(jb, ",\"right\":");
    jb_append_avl_node(jb, n->right);
    jb_append(jb, "}");
}

static void jb_append_splay_node(JsonBuf *jb, const SplayNode *n) {
    if (!n) { jb_append(jb, "null"); return; }
    jb_append(jb, "{\"id\":"); jb_append_json_str(jb, n->id);
    jb_append(jb, ",\"name\":"); jb_append_json_str(jb, n->name);
    jb_appendf(jb, ",\"hits\":%d,\"label\":\"%s (hits=%d)\",\"left\":", n->access_count, n->id, n->access_count);
    jb_append_splay_node(jb, n->left);
    jb_append(jb, ",\"right\":");
    jb_append_splay_node(jb, n->right);
    jb_append(jb, "}");
}

static void jb_append_heap_node(JsonBuf *jb, const BinaryHeap *h, int idx) {
    if (!h || idx >= h->size) { jb_append(jb, "null"); return; }
    jb_append(jb, "{\"id\":"); jb_append_json_str(jb, h->data[idx].id);
    jb_append(jb, ",\"name\":"); jb_append_json_str(jb, h->data[idx].name);
    jb_appendf(jb, ",\"key\":%.2f,\"label\":\"%s (%.0f)\",\"left\":",
               h->data[idx].key, h->data[idx].id, h->data[idx].key);
    jb_append_heap_node(jb, h, 2 * idx + 1);
    jb_append(jb, ",\"right\":");
    jb_append_heap_node(jb, h, 2 * idx + 2);
    jb_append(jb, "}");
}

static void jb_append_lcrs_node(JsonBuf *jb, const LCRSNode *n) {
    if (!n) { jb_append(jb, "null"); return; }
    jb_append(jb, "{\"label\":"); jb_append_json_str(jb, n->label);
    jb_append(jb, ",\"meta\":"); jb_append_json_str(jb, n->meta);
    jb_append(jb, ",\"left\":"); jb_append_lcrs_node(jb, n->first_child);
    jb_append(jb, ",\"right\":"); jb_append_lcrs_node(jb, n->next_sibling);
    jb_append(jb, "}");
}

static int parse_numeric_id(const char *id) {
    if (!id) return 0;
    const char *p = id;
    while (*p && !isdigit((unsigned char)*p)) p++;
    return *p ? atoi(p) : 0;
}

API_EXPORT char *engine_ds_trees_json(const char *tree_type, const char *arg) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    Date today = get_current_date();
    JsonBuf jb;
    jb_init(&jb);

    if (tree_type && strcmp(tree_type, "avl") == 0) {
        AVLNode *root = NULL;
        char rot_log[512] = "";
        for (int i = 0; i < g_inv.count; i++) {
            long days = get_days_remaining(&g_inv.items[i], today);
            root = avl_insert(root, days, g_inv.items[i].id, g_inv.items[i].name, rot_log, sizeof(rot_log));
        }
        jb_append(&jb, "{\"ok\":true,\"tree_type\":\"avl\"");
        jb_appendf(&jb, ",\"height\":%d,\"rotations\":", avl_height(root));
        jb_append_json_str(&jb, strlen(rot_log) > 0 ? rot_log : "Balanced (no rotations triggered)");
        jb_append(&jb, ",\"tree\":"); jb_append_avl_node(&jb, root);
        jb_append(&jb, "}");
        avl_free(root);
        return jb.buf;
    }

    if (tree_type && strcmp(tree_type, "splay") == 0) {
        if (arg && *arg) {
            bool hit = false;
            access_item_in_cache(&g_inv, arg, &hit);
        }
        /* Seed cache with first 4 items if empty */
        if (!g_inv.access_cache) {
            for (int i = 0; i < g_inv.count && i < 4; i++) {
                access_item_in_cache(&g_inv, g_inv.items[i].id, NULL);
            }
        }
        jb_append(&jb, "{\"ok\":true,\"tree_type\":\"splay\"");
        jb_append(&jb, ",\"root_id\":"); jb_append_json_str(&jb, g_inv.access_cache ? g_inv.access_cache->id : "");
        jb_append(&jb, ",\"root_name\":"); jb_append_json_str(&jb, g_inv.access_cache ? g_inv.access_cache->name : "Empty");
        jb_append(&jb, ",\"tree\":"); jb_append_splay_node(&jb, g_inv.access_cache);
        jb_append(&jb, "}");
        return jb.buf;
    }

    if (tree_type && (strcmp(tree_type, "heap_min") == 0 || strcmp(tree_type, "heap_max") == 0)) {
        bool is_min = (strcmp(tree_type, "heap_min") == 0);
        BinaryHeap *h = heap_create(g_inv.count + 4, is_min);
        for (int i = 0; i < g_inv.count; i++) {
            HeapEntry e;
            e.item_idx = i;
            strncpy(e.id, g_inv.items[i].id, ID_LEN - 1); e.id[ID_LEN - 1] = '\0';
            strncpy(e.name, g_inv.items[i].name, MAX_NAME_LEN - 1); e.name[MAX_NAME_LEN - 1] = '\0';
            e.days_left = get_days_remaining(&g_inv.items[i], today);
            e.key = is_min ? (double)e.days_left : g_inv.items[i].total_cost;
            heap_push(h, e);
        }
        jb_append(&jb, "{\"ok\":true,\"tree_type\":");
        jb_append_json_str(&jb, tree_type);
        jb_append(&jb, ",\"array\":[");
        for (int i = 0; i < h->size; i++) {
            if (i > 0) jb_append(&jb, ",");
            jb_append(&jb, "{\"id\":"); jb_append_json_str(&jb, h->data[i].id);
            jb_append(&jb, ",\"name\":"); jb_append_json_str(&jb, h->data[i].name);
            jb_appendf(&jb, ",\"key\":%.2f}", h->data[i].key);
        }
        jb_append(&jb, "],\"tree\":");
        jb_append_heap_node(&jb, h, 0);
        jb_append(&jb, "}");
        heap_free(h);
        return jb.buf;
    }

    if (tree_type && strcmp(tree_type, "bplus") == 0) {
        BPlusTree *bp = bplus_create();
        int min_k = 1, max_k = 20;
        if (arg && *arg) sscanf(arg, "%d,%d", &min_k, &max_k);
        if (min_k > max_k) { int t = min_k; min_k = max_k; max_k = t; }

        for (int i = 0; i < g_inv.count; i++) {
            int num = parse_numeric_id(g_inv.items[i].id);
            if (num <= 0) num = i + 1;
            bplus_insert(bp, num, g_inv.items[i].id, g_inv.items[i].name);
        }
        int r_keys[64];
        char r_ids[64][ID_LEN];
        char r_names[64][MAX_NAME_LEN];
        int r_cnt = bplus_range_search(bp, min_k, max_k, r_keys, r_ids, r_names, 64);

        jb_append(&jb, "{\"ok\":true,\"tree_type\":\"bplus\"");
        jb_appendf(&jb, ",\"order\":%d,\"count\":%d,\"min_key\":%d,\"max_key\":%d", BPLUS_ORDER, bp->count, min_k, max_k);
        jb_append(&jb, ",\"range_results\":[");
        for (int i = 0; i < r_cnt; i++) {
            if (i > 0) jb_append(&jb, ",");
            jb_appendf(&jb, "{\"key\":%d,\"id\":", r_keys[i]);
            jb_append_json_str(&jb, r_ids[i]);
            jb_append(&jb, ",\"name\":"); jb_append_json_str(&jb, r_names[i]);
            jb_append(&jb, "}");
        }
        jb_append(&jb, "],\"leaf_blocks\":[");
        const BPlusNode *leaf = bp->root;
        while (leaf && !leaf->is_leaf) leaf = leaf->children[0];
        int b_idx = 0;
        while (leaf) {
            if (b_idx++ > 0) jb_append(&jb, ",");
            jb_append(&jb, "[");
            for (int i = 0; i < leaf->num_keys; i++) {
                if (i > 0) jb_append(&jb, ",");
                jb_appendf(&jb, "{\"key\":%d,\"id\":", leaf->keys[i]);
                jb_append_json_str(&jb, leaf->ids[i]);
                jb_append(&jb, "}");
            }
            jb_append(&jb, "]");
            leaf = leaf->next_leaf;
        }
        jb_append(&jb, "]}");
        bplus_free(bp);
        return jb.buf;
    }

    if (tree_type && strcmp(tree_type, "lcrs") == 0) {
        NaryNode *root = nary_create_node("Inventory", "Root");
        char cats[MAX_BUDGETS][MAX_CATEGORY_LEN];
        NaryNode *cat_nodes[MAX_BUDGETS];
        int nc = 0;
        for (int i = 0; i < g_inv.count; i++) {
            int cidx = -1;
            for (int j = 0; j < nc; j++) {
                if (strcmp(cats[j], g_inv.items[i].category) == 0) { cidx = j; break; }
            }
            if (cidx == -1 && nc < MAX_NARY_CHILDREN) {
                cidx = nc++;
                strcpy(cats[cidx], g_inv.items[i].category);
                cat_nodes[cidx] = nary_create_node(cats[cidx], "Category");
                nary_add_child(root, cat_nodes[cidx]);
            }
            if (cidx >= 0) {
                nary_add_child(cat_nodes[cidx], nary_create_node(g_inv.items[i].name, g_inv.items[i].id));
            }
        }
        LCRSNode *lcrs = nary_to_lcrs_binary(root);
        jb_append(&jb, "{\"ok\":true,\"tree_type\":\"lcrs\",\"tree\":");
        jb_append_lcrs_node(&jb, lcrs);
        jb_append(&jb, "}");
        lcrs_free(lcrs);
        nary_free(root);
        return jb.buf;
    }

    if (tree_type && strcmp(tree_type, "threaded") == 0) {
        ThreadedNode *tbt = NULL;
        for (int i = 0; i < g_inv.count; i++) {
            tbt = tbt_insert(tbt, g_inv.items[i].total_cost, g_inv.items[i].id, g_inv.items[i].name);
        }
        char seq[2048] = "";
        tbt_inorder(tbt, seq, sizeof(seq));
        jb_append(&jb, "{\"ok\":true,\"tree_type\":\"threaded\",\"inorder_cost_sorted\":");
        jb_append_json_str(&jb, seq);
        jb_append(&jb, "}");
        tbt_free(tbt);
        return jb.buf;
    }

    /* Default: Binary Search Tree (BST) with optional delete/lca + all 5 traversals */
    BSTNode *bst = NULL;
    for (int i = 0; i < g_inv.count; i++) {
        long days = get_days_remaining(&g_inv.items[i], today);
        bst = bst_insert(bst, days, g_inv.items[i].id, g_inv.items[i].name, g_inv.items[i].total_cost);
    }

    char note_msg[128] = "BST ordered by Days Remaining (tie-broken by Item ID)";
    if (arg && strncmp(arg, "delete:", 7) == 0) {
        const char *del_id = arg + 7;
        BSTNode *found = bst_search_by_id(bst, del_id);
        if (found) {
            bst = bst_delete(bst, found->key, found->id);
            snprintf(note_msg, sizeof(note_msg), "Deleted %s from BST (0/1/2-child handling)", del_id);
        } else {
            snprintf(note_msg, sizeof(note_msg), "ID %s not found in BST", del_id);
        }
    }

    char pre[2048] = "", ino[2048] = "", post[2048] = "", lvl[2048] = "", morris[2048] = "";
    bst_preorder(bst, pre, sizeof(pre));
    bst_inorder(bst, ino, sizeof(ino));
    bst_postorder(bst, post, sizeof(post));
    bst_level_order(bst, lvl, sizeof(lvl));
    bst_morris_inorder(bst, morris, sizeof(morris));

    char lca_id[ID_LEN] = "";
    if (g_inv.count >= 2) {
        const char *id1 = g_inv.items[0].id;
        const char *id2 = g_inv.items[g_inv.count - 1].id;
        if (arg && strncmp(arg, "lca:", 4) == 0) {
            char buf[64];
            strncpy(buf, arg + 4, sizeof(buf) - 1);
            buf[sizeof(buf) - 1] = '\0';
            char *comma = strchr(buf, ',');
            if (comma) {
                *comma = '\0';
                const BSTNode *lca = bst_lca_by_ids(bst, buf, comma + 1);
                if (lca) strcpy(lca_id, lca->id);
            }
        } else {
            const BSTNode *lca = bst_lca_by_ids(bst, id1, id2);
            if (lca) strcpy(lca_id, lca->id);
        }
    }

    jb_append(&jb, "{\"ok\":true,\"tree_type\":\"bst\",\"note\":");
    jb_append_json_str(&jb, note_msg);
    jb_appendf(&jb, ",\"height\":%d,\"nodes\":%d,\"leaves\":%d,\"internal\":%d",
               bst_height(bst), bst_count_nodes(bst), bst_count_leaves(bst), bst_count_internal(bst));
    jb_append(&jb, ",\"lca_id\":"); jb_append_json_str(&jb, lca_id);
    jb_append(&jb, ",\"preorder\":"); jb_append_json_str(&jb, pre);
    jb_append(&jb, ",\"inorder\":"); jb_append_json_str(&jb, ino);
    jb_append(&jb, ",\"postorder\":"); jb_append_json_str(&jb, post);
    jb_append(&jb, ",\"level_order\":"); jb_append_json_str(&jb, lvl);
    jb_append(&jb, ",\"morris_inorder\":"); jb_append_json_str(&jb, morris);
    jb_append(&jb, ",\"tree\":"); jb_append_bst_node(&jb, bst);
    jb_append(&jb, "}");
    bst_free(bst);
    return jb.buf;
}

API_EXPORT char *engine_ds_graph_json(const char *op, const char *src, const char *dst, const char *rel) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    InventoryGraph *g = g_inv.pairing_graph;
    if (!g) return jb_status_json(false, "Graph not initialized");

    if (op && strcmp(op, "add_edge") == 0) {
        if (!graph_add_edge(g, src, dst, (rel && *rel) ? rel : "Paired")) {
            return jb_status_json(false, "Could not add edge (invalid IDs, self-loop, or already connected).");
        }
        log_activity(&g_inv, "Added pairing edge %s <-> %s", src, dst);
        jb_autosave();
    } else if (op && strcmp(op, "remove_edge") == 0) {
        if (!graph_remove_edge(g, src, dst)) {
            return jb_status_json(false, "Edge does not exist.");
        }
        log_activity(&g_inv, "Removed pairing edge %s <-> %s", src, dst);
        jb_autosave();
    }

    const char *start_id = (src && *src) ? src : (g->num_vertices > 0 ? g->vertices[0].id : "");
    const char *target_id = (dst && *dst) ? dst : (g->num_vertices > 1 ? g->vertices[g->num_vertices - 1].id : start_id);

    int bfs_ord[MAX_GRAPH_NODES], bfs_dist[MAX_GRAPH_NODES];
    int dfs_ord[MAX_GRAPH_NODES], path_ord[MAX_GRAPH_NODES], comps[MAX_GRAPH_NODES];
    int bfs_n = graph_bfs(g, start_id, bfs_ord, bfs_dist, MAX_GRAPH_NODES);
    int dfs_n = graph_dfs(g, start_id, dfs_ord, MAX_GRAPH_NODES);
    int path_n = graph_shortest_path(g, start_id, target_id, path_ord, MAX_GRAPH_NODES);
    char cycle_desc[128] = "";
    bool has_cycle = graph_has_cycle(g, cycle_desc, sizeof(cycle_desc));
    int num_comps = graph_connected_components(g, comps);

    JsonBuf jb;
    jb_init(&jb);
    jb_append(&jb, "{\"ok\":true");
    jb_appendf(&jb, ",\"num_vertices\":%d,\"edge_count\":%d,\"has_cycle\":%s,\"cycle_desc\":",
               g->num_vertices, g->edge_count, has_cycle ? "true" : "false");
    jb_append_json_str(&jb, cycle_desc);
    jb_appendf(&jb, ",\"connected_components\":%d", num_comps);

    /* Vertices */
    jb_append(&jb, ",\"vertices\":[");
    for (int i = 0; i < g->num_vertices; i++) {
        if (i > 0) jb_append(&jb, ",");
        jb_append(&jb, "{\"id\":"); jb_append_json_str(&jb, g->vertices[i].id);
        jb_append(&jb, ",\"name\":"); jb_append_json_str(&jb, g->vertices[i].name);
        jb_append(&jb, ",\"category\":"); jb_append_json_str(&jb, g->vertices[i].category);
        jb_appendf(&jb, ",\"component\":%d}", comps[i]);
    }
    jb_append(&jb, "]");

    /* Edges */
    jb_append(&jb, ",\"edges\":[");
    int ec = 0;
    for (int u = 0; u < g->num_vertices; u++) {
        GraphAdjNode *cur = g->adj_list[u];
        while (cur) {
            if (u < cur->dest) {
                if (ec++ > 0) jb_append(&jb, ",");
                jb_append(&jb, "{\"u\":"); jb_append_json_str(&jb, g->vertices[u].id);
                jb_append(&jb, ",\"v\":"); jb_append_json_str(&jb, g->vertices[cur->dest].id);
                jb_append(&jb, ",\"relation\":"); jb_append_json_str(&jb, cur->relation);
                jb_append(&jb, "}");
            }
            cur = cur->next;
        }
    }
    jb_append(&jb, "]");

    /* Adjacency Matrix */
    jb_append(&jb, ",\"adj_matrix\":[");
    for (int i = 0; i < g->num_vertices; i++) {
        if (i > 0) jb_append(&jb, ",");
        jb_append(&jb, "[");
        for (int j = 0; j < g->num_vertices; j++) {
            if (j > 0) jb_append(&jb, ",");
            jb_appendf(&jb, "%d", g->adj_matrix[i][j]);
        }
        jb_append(&jb, "]");
    }
    jb_append(&jb, "]");

    /* Adjacency List */
    jb_append(&jb, ",\"adj_list\":[");
    for (int i = 0; i < g->num_vertices; i++) {
        if (i > 0) jb_append(&jb, ",");
        jb_append(&jb, "{\"id\":"); jb_append_json_str(&jb, g->vertices[i].id);
        jb_append(&jb, ",\"neighbors\":[");
        GraphAdjNode *cur = g->adj_list[i];
        int k = 0;
        while (cur) {
            if (k++ > 0) jb_append(&jb, ",");
            jb_append_json_str(&jb, g->vertices[cur->dest].id);
            cur = cur->next;
        }
        jb_append(&jb, "]}");
    }
    jb_append(&jb, "]");

    /* BFS, DFS, Shortest Path */
    jb_append(&jb, ",\"bfs\":[");
    for (int i = 0; i < bfs_n; i++) {
        if (i > 0) jb_append(&jb, ",");
        jb_append(&jb, "{\"id\":"); jb_append_json_str(&jb, g->vertices[bfs_ord[i]].id);
        jb_append(&jb, ",\"name\":"); jb_append_json_str(&jb, g->vertices[bfs_ord[i]].name);
        jb_appendf(&jb, ",\"dist\":%d}", bfs_dist[i]);
    }
    jb_append(&jb, "],\"dfs\":[");
    for (int i = 0; i < dfs_n; i++) {
        if (i > 0) jb_append(&jb, ",");
        jb_append(&jb, "{\"id\":"); jb_append_json_str(&jb, g->vertices[dfs_ord[i]].id);
        jb_append(&jb, ",\"name\":"); jb_append_json_str(&jb, g->vertices[dfs_ord[i]].name);
        jb_append(&jb, "}");
    }
    jb_append(&jb, "],\"shortest_path\":[");
    for (int i = 0; i < path_n; i++) {
        if (i > 0) jb_append(&jb, ",");
        jb_append_json_str(&jb, g->vertices[path_ord[i]].id);
    }
    jb_append(&jb, "]}");
    return jb.buf;
}

API_EXPORT char *engine_ds_hash_json(const char *mode, const char *lookup_key) {
    if (!g_initialized) return jb_status_json(false, "Engine not initialized");
    JsonBuf jb;
    jb_init(&jb);

    const char *m = (mode && *mode) ? mode : "open_chaining";
    const char *key = (lookup_key && *lookup_key) ? lookup_key : (g_inv.count > 0 ? g_inv.items[0].id : "");

    if (strcmp(m, "open_chaining") == 0) {
        int steps = 0;
        int found_idx = g_inv.id_hash ? cht_get(g_inv.id_hash, key, &steps) : -1;
        double lf = g_inv.id_hash ? (double)g_inv.id_hash->count / (double)CHAIN_HASH_BUCKETS : 0.0;

        jb_append(&jb, "{\"ok\":true,\"mode\":\"open_chaining\"");
        jb_appendf(&jb, ",\"table_size\":%d,\"item_count\":%d,\"collisions\":%d,\"load_factor\":%.3f",
                   CHAIN_HASH_BUCKETS, g_inv.id_hash ? g_inv.id_hash->count : 0,
                   g_inv.id_hash ? g_inv.id_hash->collision_count : 0, lf);
        jb_append(&jb, ",\"lookup_key\":"); jb_append_json_str(&jb, key);
        jb_appendf(&jb, ",\"lookup_found\":%s,\"lookup_steps\":%d", found_idx != -1 ? "true" : "false", steps);
        jb_append(&jb, ",\"buckets\":[");
        for (int b = 0; b < CHAIN_HASH_BUCKETS; b++) {
            if (b > 0) jb_append(&jb, ",");
            jb_appendf(&jb, "{\"bucket\":%d,\"chain\":[", b);
            ChainNode *cur = g_inv.id_hash ? g_inv.id_hash->buckets[b] : NULL;
            int k = 0;
            while (cur) {
                if (k++ > 0) jb_append(&jb, ",");
                jb_append(&jb, "{\"key\":"); jb_append_json_str(&jb, cur->key);
                jb_append(&jb, ",\"name\":"); jb_append_json_str(&jb, cur->label);
                jb_appendf(&jb, ",\"index\":%d}", cur->item_index);
                cur = cur->next;
            }
            jb_append(&jb, "]}");
        }
        jb_append(&jb, "]}");
        return jb.buf;
    }

    ProbeMode pm = PROBE_LINEAR;
    if (strcmp(m, "quadratic") == 0) pm = PROBE_QUADRATIC;
    else if (strcmp(m, "double") == 0) pm = PROBE_DOUBLE_HASH;

    OpenHashTable oht;
    oht_init(&oht, pm);
    for (int i = 0; i < g_inv.count; i++) {
        oht_insert(&oht, g_inv.items[i].id, g_inv.items[i].name, i);
    }

    int probe_seq[OPEN_HASH_SIZE];
    int seq_len = 0;
    int found = oht_search(&oht, key, probe_seq, OPEN_HASH_SIZE, &seq_len);
    double lf = (double)oht.count / (double)OPEN_HASH_SIZE;

    jb_append(&jb, "{\"ok\":true,\"mode\":"); jb_append_json_str(&jb, m);
    jb_appendf(&jb, ",\"table_size\":%d,\"item_count\":%d,\"collisions\":%d,\"total_probes\":%d,\"load_factor\":%.3f",
               OPEN_HASH_SIZE, oht.count, oht.total_collisions, oht.total_probes, lf);
    jb_append(&jb, ",\"lookup_key\":"); jb_append_json_str(&jb, key);
    jb_appendf(&jb, ",\"lookup_found\":%s,\"probe_sequence\":[", found != -1 ? "true" : "false");
    for (int i = 0; i < seq_len; i++) {
        if (i > 0) jb_append(&jb, ",");
        jb_appendf(&jb, "%d", probe_seq[i]);
    }
    jb_append(&jb, "],\"slots\":[");
    for (int s = 0; s < OPEN_HASH_SIZE; s++) {
        if (s > 0) jb_append(&jb, ",");
        jb_appendf(&jb, "{\"slot\":%d,\"occupied\":%s", s, oht.slots[s].state == SLOT_OCCUPIED ? "true" : "false");
        if (oht.slots[s].state == SLOT_OCCUPIED) {
            jb_append(&jb, ",\"key\":"); jb_append_json_str(&jb, oht.slots[s].key);
            jb_append(&jb, ",\"name\":"); jb_append_json_str(&jb, oht.slots[s].label);
            jb_appendf(&jb, ",\"home\":%d", oht.slots[s].home_bucket);
        }
        jb_append(&jb, "}");
    }
    jb_append(&jb, "]}");
    return jb.buf;
}

API_EXPORT char *engine_get_concepts_json(void) {
    JsonBuf jb;
    jb_init(&jb);
    jb_append(&jb, "{\"ok\":true,\"course\":\"CS233AI - Data Structures (RVCE Sem III)\",\"concepts\":[");
    const char *rows[][4] = {
        {"Unit I", "ADT & Dynamic Memory Allocation", "Inventory, Item, Date, CategoryBudget ADTs; malloc/realloc/calloc/free across all modules", "common.h, inventory.c, ds_linear.c"},
        {"Unit I", "Doubly Linked List & Merge Sort", "Primary dynamic item list traversal (forward/backward), iterative & recursive reverse, split halves, O(N log N) Merge Sort", "ds_linear.c (DoublyLinkedList)"},
        {"Unit I", "Singly Linked List & Floyd Cycle Check", "Watchlist traversal, iterative/recursive reversal, Tortoise & Hare cycle detection", "ds_linear.c (sll_detect_cycle)"},
        {"Unit I", "Circular Linked List & Sparse Matrix", "Round-robin inspection rotation & Josephus audit schedule; Category x 12-Month wastage Sparse Matrix triplets", "ds_linear.c, analytics.c"},
        {"Unit II", "Linked Undo/Redo Stacks & MinMax Stack", "Multi-level Undo and Redo history stacks; O(1) Min/Max cost tracking stack", "ds_linear.c, inventory.c"},
        {"Unit II", "Parenthesis Balance, Infix->Postfix & Hanoi", "Formula/Budget Expression Evaluator using LIFO stack + Iterative Stack Tower of Hanoi rack solver", "ds_linear.c"},
        {"Unit III", "Circular Array Queue & Deque", "O(1) Circular Queue audit trail buffer (200 logs); Double-Ended Queue prioritizing urgent vs routine restocking", "ds_linear.c (CircularLogQueue, Deque)"},
        {"Unit III", "Linked Queue & Dual-Structure Adapters", "BFS traversal queue, Stack using 2 Queues (Part A), Queue using 2 Stacks (Part A)", "ds_linear.c"},
        {"Unit IV", "BST, Traversals, Metrics & Morris", "Expiry-keyed BST (insert/delete 0-1-2 children), Pre/In/Post/Level-Order/Morris Inorder, Height, Depth, Leaf/Internal counts, LCA", "ds_trees.c (BSTNode)"},
        {"Unit IV", "Expression Tree, N-ary->Binary & Threaded BST", "Arithmetic Expression Tree evaluator, N-ary Category->Item LCRS Binary Tree, Inorder Threaded BST", "ds_trees.c"},
        {"Unit V", "Binary Heap (Min/Max) & Heap Sort", "FEFO Min-Heap for soonest expiring items, Max-Heap for Top-K wastage/cost, O(N log N) Heap Sort", "ds_trees.c, analytics.c"},
        {"Unit V", "AVL, Splay, Trie & B+ Tree", "AVL self-balancing rotations (LL/RR/LR/RL), Splay Tree access cache, Trie prefix autocomplete, Order-4 B+ Tree range index", "ds_trees.c"},
        {"Unit V", "Graphs (Matrix + List, BFS, DFS, Shortest Path)", "Item pairing & recipe dependency graph with cycle detection & connected components", "ds_graph_hash.c, storage.c"},
        {"Unit V", "Open & Closed Hashing", "Separate Chaining O(1) Item ID index + Linear/Quadratic/Double probing collision inspector", "ds_graph_hash.c, inventory.c"}
    };
    int n = (int)(sizeof(rows) / sizeof(rows[0]));
    for (int i = 0; i < n; i++) {
        if (i > 0) jb_append(&jb, ",");
        jb_append(&jb, "{\"unit\":"); jb_append_json_str(&jb, rows[i][0]);
        jb_append(&jb, ",\"topic\":"); jb_append_json_str(&jb, rows[i][1]);
        jb_append(&jb, ",\"usage\":"); jb_append_json_str(&jb, rows[i][2]);
        jb_append(&jb, ",\"file\":"); jb_append_json_str(&jb, rows[i][3]);
        jb_append(&jb, "}");
    }
    jb_append(&jb, "]}");
    return jb.buf;
}
