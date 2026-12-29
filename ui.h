#ifndef UI_H
#define UI_H

#include "common.h"

#define COLOR_DEFAULT 7
#define COLOR_SAFE 10
#define COLOR_WARNING 14
#define COLOR_CRITICAL 12
#define COLOR_EXPIRED 4
#define COLOR_HEADER 15
#define COLOR_INFO 11
#define COLOR_FAVORITE 13

void set_color(int color);

void clear_screen(void);

void print_banner(const char *title);

void press_any_key(void);

void get_string_input(const char *prompt, char *dest, size_t max_len);
int get_int_input(const char *prompt, int min_val, int max_val);
double get_double_input(const char *prompt, double min_val, double max_val);
Date get_date_input(const char *prompt);
Date get_date_input_or_default(const char *prompt, Date default_val);

void print_item_row(const Item *item, int index, Date ref_date);
void display_inventory(const Inventory *inv, Date ref_date);
void display_dashboard(const Inventory *inv, Date ref_date);
void display_expiry_cost_analysis(const Inventory *inv, Date ref_date);
void display_category_spending(const Inventory *inv);
void display_activity_logs(const Inventory *inv);

#endif
