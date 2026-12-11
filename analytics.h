#ifndef ANALYTICS_H
#define ANALYTICS_H

#include "common.h"
#include "ds_linear.h"
#include "ds_trees.h"

typedef struct {
    double total_value;             /* Net Stock Value (Cost) */
    double net_stock_value_retail;  /* Net Stock Value (Retail) */
    double total_spent;             /* Total Purchase Spend */
    double net_revenue;             /* Net Sales Revenue */
    double cogs;                    /* Cost of Goods Sold */
    double total_consumed;          /* Internal Consumption Cost */
    double total_amount_used;       /* COGS + Consumption Cost */
    double total_wasted;            /* Realized Wastage Cost (logged + expired) */
    double at_risk_value;           /* Critical + Warning stock value */
    double wastage_pct;             /* Wastage Cost / Total Purchase Spend * 100 */
    double gross_profit;            /* Net Revenue - COGS */
    double net_operating_profit;    /* Gross Profit - Realized Wastage */
    double gross_margin_pct;
    double net_margin_pct;
    int expired_count;
    int near_expiry_count;
    int critical_count;
    int warning_count;
    int safe_count;
    int low_stock_count;
    int dead_stock_count;
} DashboardStats;

DashboardStats calculate_dashboard_stats(const Inventory *inv, Date ref_date);
void analyze_categories(const Inventory *inv, double *cat_spending, double *cat_wastage, char categories[][MAX_CATEGORY_LEN], int *num_categories);
void analyze_monthly_spending(const Inventory *inv, int target_year, double monthly_totals[12]);

/* Binary Heap (FEFO Min-Heap / Cost & Waste Max-Heap) Top-K Extractors */
int get_top_k_fefo(const Inventory *inv, int k, Date ref_date, HeapEntry *out_entries);
int get_top_k_wasted(const Inventory *inv, int k, Date ref_date, HeapEntry *out_entries);
int get_top_k_expensive(const Inventory *inv, int k, HeapEntry *out_entries);
int get_top_k_profitable(const Inventory *inv, int k, Date ref_date, HeapEntry *out_entries);

/* Unit I: Sparse Matrix of Category x 12 Months Wastage */
SparseMatrix *build_waste_sparse_matrix(const Inventory *inv, Date ref_date, char categories[][MAX_CATEGORY_LEN], int *num_categories);

void print_most_wasted_items(const Inventory *inv, int limit);
void print_most_expensive_items(const Inventory *inv, int limit);
void print_soonest_expiring_items(const Inventory *inv, int limit, Date ref_date);
void print_low_stock_alerts(const Inventory *inv);
bool calculate_depletion_date(const Item *item, Date ref_date, Date *depletion_date, long *days_left);

#endif /* ANALYTICS_H */
